# R15 — Optional `.bec` bytecode pipeline/loader (experimental)

- **ID:** r15-bytecode-pipeline-loader
- **Status:** done (PR opened, CI green; hardware benchmark pending / merge human)
- **Created:** 2026-12-04
- **Approved:** 2026-12-04 (user, clarify-feature same-pass approval; pre-approved for implementation/PR flow; merge remains human)
- **Source/links:**
  - Umbrella: [`../needs-clarification/r15-r16-r17-experimental-bytecode-ui-solidification.md`](../needs-clarification/r15-r16-r17-experimental-bytecode-ui-solidification.md)
  - Consolidated plan: [`../consolidated-improvement-plan.md`](../consolidated-improvement-plan.md) (R15, P2, not started)
  - History: [`../../history/2026-11-04-after-ts-optimizations.md`](../../history/2026-11-04-after-ts-optimizations.md)
  - Related idea (bytecode persistence, naming collision): [`../../ideas/2026-11-09-new-ideas.md`](../../ideas/2026-11-09-new-ideas.md) — "R24 — Berry bytecode (`.bec`) persistence..." is **not** consolidated-plan R24 HTTP server (`./r24-berry-script-http-server-api.md`). This R15 item is the canonical reconciled bytecode experiment; do not cross-link to HTTP R24 for bytecode semantics.
  - Berry runtime/load paths: `components/berry_lang/src/berry_runtime.cpp` (`read_virtual_file`, `compile_and_release_source`, `berry_runtime_run_file`, `native_cos_import`), `components/shell/src/shell_script.c`, `components/shell/src/shell_berry_cmd.c`
- **Approval:** Approved by user on 2026-12-04 during clarify-feature after specification review. Pre-approved for implementation/PR/babysit-to-green flow; merge remains a human action. Default benchmark baselines in acceptance criteria confirmed as written.

## Summary

Benchmark-gated experiment: add an **optional** `.bec` bytecode pipeline/loader for Berry scripts. Source (`.be`/TS-compiled Berry source) remains supported and authoritative. Bytecode is an opt-in deployment/cache artifact with version/compatibility checks and automatic safe fallback to source on mismatch/corruption/read failure.

## Scope

- **In scope (v1 experiment):**
  - Define opt-in configuration for bytecode persistence/loading (build-time and/or runtime flash config; exact mechanism finalized before implementation, default: off).
  - Add bytecode save/load integration for selected load paths where safe and measurable: at minimum `berry_runtime_run_file` / app/script execution path; evaluate `native_cos_import` relative-module path as part of same reconciled design (include or explicitly defer with rationale in implementation PR).
  - Freshness/validity policy: prefer valid `.bec` only when compatible with pinned Berry/format version and not stale/corrupt; otherwise compile from source and optionally regenerate `.bec` when enabled.
  - Version/compatibility tracking: bytecode artifact must be tied to pinned Berry bytecode format/version (and any COS-relevant config/version salt decided in design) so incompatible artifacts never execute.
  - Automatic safe fallback: any load/read/verify/version/decode failure falls back to source compilation path with clear log/diagnostic; no crash, no undefined behavior.
  - Benchmark/evidence report under `docs/reports/` with before/after measurements and pass/fail conclusions.
- **Non-goals:**
  - No removal/change of source-authoritative workflow; `.bec` is optional.
  - No general dynamic TS app solidification and no firmware-bundled solidification (R17).
  - No UI allocation policy changes (R16).
  - No silent semantic/behavior changes in script execution.
  - No divergent bytecode implementations across load paths; one reconciled design.
  - No claim of memory/startup win without target-hardware evidence.

## Acceptance criteria / definition of done

- [ ] **Design/spec finalized in PR/ready item:** opt-in config mechanism, freshness rule, version/compatibility scheme, save/load locations, and load-path coverage (`run_file`/app path; `native_cos_import` decision explicit) documented.
- [ ] **Correctness:** With feature off, behavior unchanged. With feature on, scripts/apps produce equivalent observable behavior to source path for tested cases.
- [ ] **Safe fallback:** Missing/stale/incompatible/corrupt/unreadable `.bec` falls back to source compilation; failure is logged clearly; no crash/hang/data corruption.
- [ ] **Versioning:** Bytecode format/version compatibility is checked before execution; incompatible artifacts are rejected and not executed.
- [ ] **Benchmarks (target HW):** On ESP32-2432S028R (CYD), ESP-IDF v6.1, record firmware image/commit/config. Compare source vs bytecode on representative cases (minimum: `autoexec`, one command script, one UI app where feasible). Measure startup/load time, heap free, largest block, min watermark during load/run, and flash/storage impact. Record exact method/commands.
- [ ] **Pass/fail baseline (default, confirm at approval):** no correctness regression; no crash; fallback verified by forced bad/missing `.bec` case; heap min watermark and largest-block regressions >10% or load-time regression >10% require explicit justification and acceptance before merge; any flash/storage increase documented. (If measurements show no meaningful win, experiment may be closed as "no-go" with evidence, no merge of risky behavior.)
- [ ] **Validation:** Scope-appropriate checks pass per `AGENTS.md` (`make format-check`, `make test`; firmware build/lint as applicable; docs checks if docs touched). Hardware/manual benchmark evidence recorded.
- [ ] **Docs/evidence:** Report in `docs/reports/` includes environment/commit/config, exact steps/commands, raw before/after numbers, and pass/fail conclusion. Consolidated plan/umbrella links updated.

## Validation plan

- **Automated (required as applicable):** `make format-check`; `make test`; `make build` and `make lint` when firmware/C-C++ touched and ESP-IDF env available; `make docs-check` when docs/Doxygen affected.
- **Hardware/manual (required for acceptance):** CYD/ESP32 benchmark run per acceptance criteria. Capture serial/log evidence, heap metrics, timing method, and artifact sizes. Include at least one forced-fallback case (missing/corrupt/incompatible `.bec`).
- **Evidence format:** Markdown report in `docs/reports/<date>-r15-bytecode-benchmark.md` (or similar) with commit, config, commands, raw numbers table, and pass/fail.

## Expected areas/files (rough)

- `components/berry_lang/src/berry_runtime.cpp` — load/compile/save/fallback integration.
- `components/berry_lang/include/berry_runtime.h` — public/runtime API changes if needed.
- `components/shell/src/shell_script.c`, `components/shell/src/shell_berry_cmd.c` — script/app load-path alignment if needed.
- `components/berry_lang/CMakeLists.txt` / Kconfig / `sdkconfig.defaults` — opt-in config.
- `storage/` or VFS paths — `.bec` artifact placement/freshness rules (design-dependent).
- `docs/reports/` — benchmark evidence.
- Tests: host/unit where feasible for fallback/version logic; hardware/manual for runtime/memory.

## Dependencies / prerequisites

- Pinned Berry version/bytecode format (current bundled Berry in `components/berry_lang` / build config). Any Berry upgrade requires bytecode compatibility review.
- R5/R2 memory instrumentation patterns useful for evidence (not a hard code dependency, but follow measurement discipline).
- Reconciliation with bytecode-persistence idea in `docs/ideas/2026-11-09-new-ideas.md` (naming collision noted above) — this item is canonical.
- Hardware access to CYD/ESP32 for meaningful benchmark acceptance.

## Risks / constraints

- **Bytecode incompatibility:** Berry version/config changes can invalidate `.bec`; must version-check and fallback.
- **Flash wear/storage:** `.bec` write-on-load may increase flash writes; opt-in and placement policy must be considered.
- **No guaranteed win:** on small scripts, overhead may outweigh benefit; experiment may end no-go.
- **Memory peak behavior:** save/load may introduce temporary buffers; measure largest block/min watermark, not only free heap.
- **Security/safety:** never execute unverified incompatible bytecode; fallback path must be robust.
- **Scope creep:** keep separate from R16/R17 and from solidification.

## Open questions

- None.

## Progress / evidence

- 2026-12-04: split candidate drafted from `r15-r16-r17-experimental-bytecode-ui-solidification.md` per clarify-feature (user chose R15-first split, same-pass approval). Ready-contract fields filled as candidate; pending explicit approval.
- 2026-12-04: user explicitly approved R15 as Ready (same pass, clarify-feature). Status set to ready, approval recorded (pre-approved for implementation/PR flow; merge remains human), moved to `docs/plan/ready/r15-bytecode-pipeline-loader.md`.
- 2026-12-05: implementation started on `feat/r15-bytecode-pipeline-loader` from `origin/main` `833f299` (main CI run 47511967872 for that commit was in progress at baseline check; PR #127 checks were green before merge).
- 2026-12-05: implemented opt-in R15 v1 (default off): `CONFIG_COS_BERRY_BYTECODE_CACHE` Kconfig; `berry_conf.h` gates `BE_USE_BYTECODE_SAVER/LOADER` on config; `berry_runtime_run_file()` loads fresh sibling `.bec` (mtime >= source, resolved real paths) and falls back to source on load failure; successful source compile saves `.bec` best-effort. Berry loader enforces magic+bytecode version (pinned Berry, bytecode v4). No COS salt in v1.
- 2026-12-05: `native_cos_import()` bytecode load/save wiring explicitly deferred for R15 v1 (rationale: keep minimal/risk-bounded; import path still compiles source unchanged; same format/helpers apply for follow-up). Documented in report/PR.
- 2026-12-05: host unit test added for path/freshness decision logic (`test/test_berry_bytecode_cache.cpp`). Hardware benchmark on CYD NOT RUN (no device in agent session) - guide/template: [`docs/reports/2026-12-05-r15-bytecode-benchmark.md`](../../reports/2026-12-05-r15-bytecode-benchmark.md).
