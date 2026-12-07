# R19 — In-browser COS simulator (Berry WASM)

- **ID:** r19-in-browser-cos-simulator
- **Status:** done (Stage 0 evidence complete on 2026-12-07; PR #132 open, CI green; pending human review/merge)
- **Created:** 2026-11-15
- **Updated:** 2026-12-07
- **Source/links:** [`plan/consolidated-improvement-plan.md`](../consolidated-improvement-plan.md) (R19, P3/M10), [`history/2026-11-05-in-browser-cos-simulator.md`](../../history/2026-11-05-in-browser-cos-simulator.md), PR [#127](https://github.com/gallayl/cos/pull/127)
- **Approval:** approved by user (2026-12-04, clarify-feature session) after Stage 0 specification; pre-approved for implementation/PR flow (merge remains human).

## Summary
Staged effort (per history spec): pin Berry revision/config parity with firmware, build reproducible Berry WASM, run VM in a dedicated Worker with watchdog/termination/recovery, define a COS platform abstraction seam and canvas renderer, and integrate into the IDE with explicit capability labels. Simulator is application-level (not ESP32/FreeRTOS/peripheral emulation) and must not claim hardware validation.

**Stage 0 (toolchain/parity spike) scaffold was delivered/merged in PR #127** (`tools/berry-wasm/`, Make targets, Node smoke harness, report). Build+smoke evidence was executed on 2026-12-07 (emsdk 3.1.74) with small scoped fixes recorded in the report; pending PR/merge. No later stage is specified as ready.

## Current context (reviewed)
- Consolidated plan lists R19 as P3/not started; no Berry WASM runtime, simulator Worker, platform abstraction backend, renderer, or simulator UI found in repo.
- History spec: [`docs/history/2026-11-05-in-browser-cos-simulator.md`](../../history/2026-11-05-in-browser-cos-simulator.md).
- Berry pinned in firmware/host builds at revision `65fce31732a9bdb91cb42cfc86e2b40f16c57514` (`components/berry_lang/CMakeLists.txt`, `test/CMakeLists.txt`); firmware config is `components/berry_lang/berry_conf.h`.

## Decisions (recorded)
- 2026-11-20 (clarify-feature, user): selected Stage 0 (toolchain/parity spike) and accepted suggested defaults for acceptance/fidelity, tooling/repro/ownership, and perf/UX/blockers.
- 2026-12-04 (clarify-feature, user): accepted Stage 0 deliverable shape: dedicated `tools/berry-wasm/` (or equivalent scripts under that area) + Makefile/script entrypoint; outputs to gitignored `build/berry-wasm/` (or equivalent build dir); no committed WASM binary; smoke harness is a small Node.js script that loads the built module and runs a trivial Berry snippet.
- 2026-12-04 (clarify-feature, user): accepted Emscripten pinning policy: build config pins an exact emsdk/Emscripten version variable (no "latest"); implementer selects a current stable version at implementation time and records the exact chosen version in the spec/report before merge; build fails with a clear message when the required toolchain is missing/mismatched as feasible.
- 2026-12-04 (clarify-feature, user): explicit approval to move Stage 0 slice to `plan/ready/`.

## Stage 0 ready slice

### Scope
- Add a reproducible Berry WASM build spike for the pinned Berry revision used by firmware.
- Provide a Makefile/script entrypoint and a small Node.js smoke harness that initializes/runs a trivial Berry snippet against the built artifact.
- Record exact tool versions, commands, outputs, and parity inputs in a dated report.

### Non-goals
- No COS platform abstraction seam, renderer, browser canvas, IDE integration, or Worker runtime productization (beyond the minimal smoke harness needed to prove the build).
- No ESP32/FreeRTOS/peripheral emulation and no hardware-validation claim.
- No committed WASM binaries by default; no CI job required for this spike.
- No Berry source behavior changes unless strictly required for the WASM build and explicitly documented.

### Acceptance criteria / definition of done
- [ ] Build scripts/config exist under `tools/berry-wasm/` (or equivalent dedicated path in that area) and expose a documented command/Makefile target to build Berry WASM.
- [ ] Build uses pinned Berry revision `65fce31732a9bdb91cb42cfc86e2b40f16c57514` and records the firmware config/parity inputs used (`components/berry_lang/berry_conf.h` and any intentional deltas documented).
- [ ] Build config pins an exact Emscripten/emsdk version (no floating "latest"); the exact chosen version is recorded in docs/report before merge.
- [ ] Build outputs go to a gitignored build directory (e.g. `build/berry-wasm/`); no generated WASM artifacts are committed.
- [ ] A Node.js smoke harness runs the built module and executes a trivial Berry snippet (e.g. arithmetic/print equivalent) with recorded pass/fail output.
- [ ] A dated report in `docs/reports/` records environment/OS, tool versions (Node, Emscripten/emsdk), Berry rev/config inputs, commands run, artifact location, smoke result, and known limitations.
- [ ] Docs label the result as Stage 0 toolchain/parity spike only: not hardware-validated, no ESP32/FreeRTOS/peripheral emulation, no COS UI/platform capability parity claimed.
- [ ] Validation evidence is recorded (commands + outcomes) per `AGENTS.md` for touched files.

## Validation plan
- Automated/local (required):
  - Run the new Berry WASM build command/Makefile target; pass.
  - Run the Node.js smoke harness against the built artifact; pass with recorded output.
  - Run `make format-check` and `make test` as baseline repo checks (no C/C++ behavior change expected; still run/report per `AGENTS.md`).
  - If frontend files are touched (not expected for Stage 0), also run frontend checks per `AGENTS.md`.
- Manual:
  - Confirm report includes exact versions/commands and explicit "not hardware-validated / no platform parity" labeling.
- Hardware/on-device:
  - Not applicable (explicitly not a hardware validation). Do not claim device/CYD validation.

## Expected areas/files (rough)
- `tools/berry-wasm/` (new: build script/config, smoke harness, README/usage as needed)
- `Makefile` (optional convenience target wiring)
- `.gitignore` (ignore build output dir if needed)
- `docs/reports/2026-12-XX-r19-stage0-berry-wasm-spike.md` (new evidence/report; date set at implementation)
- `docs/plan/ready/r19-in-browser-cos-simulator.md` (this item; move to `done/` when delivered with evidence)
- `docs/plan/consolidated-improvement-plan.md` (cross-link/status update)

## Dependencies / prerequisites
- Pinned Berry source revision `65fce31732a9bdb91cb42cfc86e2b40f16c57514` and access to firmware Berry config (`components/berry_lang/berry_conf.h`).
- Emscripten/emsdk installed at the exact version pinned by the slice.
- Node.js available for the smoke harness.
- Local build environment able to run repo baseline checks (`make format-check`, `make test`) per `AGENTS.md`.

## Risks / constraints
- Berry config/feature drift between firmware and WASM build can invalidate parity claims; any delta must be explicit.
- Emscripten/toolchain differences may require small build shims; avoid patching vendored/pinned Berry sources unless unavoidable and documented.
- Artifact reproducibility depends on pinned tool versions and documented commands.
- P3/XL overall effort remains staged; this slice proves only build/toolchain feasibility.

## Open questions / blocker
- **Open questions:** none for this Stage 0 slice.
- **Scope gate:** no later simulator stage is specified/approved as ready. Promote only a separately specified/approved slice.

## Progress / evidence
- 2026-11-15: created (XL, staged; scoping/decisions required).
- 2026-11-15: reviewed R19 needs-clarification, consolidated plan (R19), and `docs/history/2026-11-05-in-browser-cos-simulator.md`; recorded gaps and asked focused clarification questions in chat (fallback after `question` tool error). Item remained in `needs-clarification` pending user answers.
- 2026-11-20 (clarify-feature, user): selected Stage 0 (toolchain/parity spike) and accepted suggested defaults for acceptance/fidelity, tooling/repro/ownership, and perf/UX/blockers. Open questions cleared; item remained needs-clarification pending promotion to a fully specified, explicitly approved ready slice.
- 2026-12-04 (clarify-feature, user): confirmed deliverable shape (`tools/berry-wasm/`, gitignored `build/berry-wasm/`, Node smoke harness, no committed WASM/CI) and Emscripten pinning policy (exact version pinned in build config; chosen version recorded before merge). Drafted Stage 0 ready-slice spec; user explicitly approved moving to `plan/ready/`.
- 2026-12-04: moved to `docs/plan/ready/r19-in-browser-cos-simulator.md` as approved ready slice (implementation not started). Consolidated plan updated.
- 2026-12-05 (Stage 0 implementation attempt, branch `feat/r19-berry-wasm-stage0`, base `origin/main@ff01376`): added `tools/berry-wasm/` build script (`build.ps1`, pinned emsdk 3.1.74, pinned Berry rev + firmware conf/coc/patch parity), `wasm_shim.c`, Node smoke harness (`smoke.mjs`), README, Make targets (`berry-wasm`, `berry-wasm-smoke`), and report `docs/reports/2026-12-05-r19-stage0-berry-wasm-spike.md`. Validation: `make format-check` PASS; `make test` first run FAIL on known intermittent Windows flake `test_berry_http_logic` exit 0xc0000139 (18/18 direct rerun PASS, full ctest rerun 34/34 PASS). Build script run confirms clear missing-toolchain message (emcc/emsdk 3.1.74 not installed in env). **Blocker:** emsdk 3.1.74 not installed here, so `make berry-wasm` build and Node smoke could not be executed; acceptance evidence for build+smoke remains pending on a machine with emsdk 3.1.74 activated. No WASM binaries committed; no hardware validation claimed.
- 2026-12-05 (PR [#127](https://github.com/gallayl/cos/pull/127) merged, `833f299`): Stage 0 scaffold delivered in `main`. Item remained in `ready/` but is not implementable now because required build+smoke evidence is blocked by missing emsdk 3.1.74 in this environment and no later stage is specified/approved. Moved to `docs/plan/needs-clarification/` as a doc-state reconciliation (no new feature scope).
- 2026-12-07 (branch `docs/r19-stage0-emsdk-evidence`, emsdk 3.1.74 at `E:\dev\emsdk`): ran build+smoke successfully. `build.ps1` PASS (built `build/berry-wasm/berry.js`+`.wasm`, gitignored); `node tools/berry-wasm/smoke.mjs build/berry-wasm/berry.js` PASS (`SMOKE_RESULT=42`, `PASS: berry_eval returned 0`). Required small scoped fixes: `build.ps1` PS5.1 include-array quoting, `wasm_shim.c` missing `string.h`/undeclared `be_dumpstack`, `smoke.mjs` Berry `raise` statement syntax -> `assert()`. `make format-check` PASS. Report updated. Not hardware-validated; no ESP32/FreeRTOS/peripheral emulation; no COS UI/platform parity claimed.
